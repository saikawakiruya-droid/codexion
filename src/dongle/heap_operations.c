#include "codexion.h"

int	heap_push(t_heap *heap, t_request request)
{
	if (heap->size >= heap->capacity)
		return (1);
	heap->data[heap->size] = request;
	heap->size++;
	heap_sift_up(heap, heap->size - 1);
	return (0);
}

/*
** Remove the request of coder `id` wherever it is in the heap: move the
** last element into its slot and restore the heap property both ways.
*/
void	heap_remove(t_heap *heap, int id)
{
	int	i;

	i = 0;
	while (i < heap->size && heap->data[i].id != id)
		i++;
	if (i >= heap->size)
		return ;
	heap->size--;
	if (i == heap->size)
		return ;
	heap->data[i] = heap->data[heap->size];
	heap_sift_down(heap, i);
	heap_sift_up(heap, i);
}
